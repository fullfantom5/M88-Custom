// ---------------------------------------------------------------------------
//	M88-Custom: where the ROMs are read from (machine presets)
//	A machine preset can have its own ROM folder (bios\<model>\). Each ROM is read from that
//	folder when it's there, else from the current folder (the shared bios folder), as M88
//	always did. With no model folder set, nothing changes.
// ---------------------------------------------------------------------------

#pragma once

namespace ROMDir
{
	// dir: the model's ROM folder, or 0 / "" for none
	void SetModelDir(const char* dir);
	const char* GetModelDir();

	// true when the model folder has this file
	bool InModel(const char* name);

	// the path to open: the model folder's copy if it has one, else the bare name
	const char* Path(const char* name);

	// the extension ROMs E1.rom to E8.rom belong to add-ons: the finder gives the file to read as En.rom
	// (false: none). Without one they're read as the other ROMs are
	void SetERomFinder(bool (*finder)(int n, char* path, int size));
	bool FindERom(int n, char* path, int size);
}
